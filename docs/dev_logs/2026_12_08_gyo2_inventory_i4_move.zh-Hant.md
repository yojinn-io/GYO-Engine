# 2026-12-08 物品的搬動：一個漏斗、請求與冪等、背包裡的可見性（`v8-arch-gyo2-inventory-i4-move`）

Owner：Object_FPS_PVP（GYO2 主會話開的 I4-move 任務卡）。分支 `claude/gyo2-inventory-i4-move-d32aa4`（開向 `gyo2`，draft PR #450）。模型／檔位：實作 Opus／high（實際 Opus 5.5）；設計審查 Opus／high（general-purpose）；純粹 Code Review Fable／high（`pure-code-reviewer`）。

## 為什麼

背包 I4 統合（`inventory-i4-integration-declaration.zh-Hant.md`）的 S11（請求與冪等）、S6′（手上的武器被搬走）、S8′／S12 的一半（容器的內容誰看得到）、S9′（`PlanPickup` 照樹放）。I4-data（#432）把玩家身上做成一棵樹，本批讓樹裡的東西動起來：撿起、搬、拆疊、丟下都經權威的同一個 System。使用者在本卡答宣告第 9.1 節兩題，原話「照建議」（Q1＝B：換彈先拿身上格子裡的、再拿背包裡的；Q2＝A：全部 high），之後「照建議，開工」。

## 經過

宣告：[inventory-i4-move-declaration.zh-Hant.md](../architecture/target/v2/inventory-i4-move-declaration.zh-Hant.md)（修訂 3）。

- 第 1～4 步一個 commit（`c00ccbc83`）：`PlanPickup` 的樹、漏斗、S6′、可見性與 Client 互相依賴（漏斗要樹才能放進背包，可見性要漏斗才有背包裡的件）。
- 第 5 步：相關突變、核心 PvP 改前改後、設計審查、純粹 Code Review、本紀錄、L1。

## 做了什麼

### 第 1 步 `PlanPickup` 照樹

- `HeldEntry::in`（件在哪個容器裡，0＝holder 自己）；`HeldEntries` 沿 `HeldItems` 遞迴；`PlacesInOrder` 列出所有位置：角色的格，再照前序走穿戴的容器。
- 放的順序（修訂 2）：一個 holder 一個 holder 來——先補這個 holder 同種的疊、再放空格，放不完才輪到下一個容器。口袋有空位時不碰背包裡的疊。
- 層數：`PlanPickup` 收件的子樹高度，放下去會超過 `kMaxCarriedDepth` 的位置跳過。
- `CarriedPlacer`（商人、倉庫頁）用同一個 `PlanPickup` 走存檔的樹。

### 第 2 步 請求與漏斗

- `ItemRequest`／`ItemRequestResult`（codec 第 1 版，欄位定長；不認得的 op 或拒絕原因讀取失敗）。
- `ItemRequestLedger`：每個使用者最近 256 個編號與結果（先進先出）；`inbox`（等著做的請求）與 `outbox`（等著送的結果）。
- `MoveItems` 取代 `PickUpItems`（FixedUpdate/PostUpdate，`JudgeInteractions` 之後）：這一步的 E 與 `inbox` 的請求照 actor 的 id 由小到大，同一個 actor 先 E 再請求。一步之內的位置由 `OwnTree`（每個 actor 一棵）與 step 層級的帳（拿走的、刪掉的、新生的、數量）追蹤。
- 拒絕原因：`NoPlayer`、`NotPlaying`、`NotAlive`、`Gone`、`OutOfReach`、`NoSuchSlot`、`WrongKind`、`Cycle`、`TooDeep`、`BadCount`、`SlotTaken`。
- 丟下：`ground_item_rules.json` 第 2 版加 `drop_distance`（出貨 0.6 m，必填，進 `rulesDigest`）；前方碰牆或超出場地放腳下，往下找第一個面。

### 第 3 步 S6′ 與換彈

- 手上的武器被搬走或丟下：呼叫 #384 的 `BeginChange` 換到預設武器，`SwitchWeapons` 原有的「手上沒有武器＝收槍時間 0」接上。
- `RoundStacks` 照 `PlacesInOrder` 的順序找子彈（Q1＝B）。

### 第 4 步 可見性與 Client

- `ShowPlayers`：容器裡的件，最外層 holder 不是這個 Peer 的玩家就 `Hide`（地上的容器的內容誰都看不到）；私人資料（`Magazine`、`Stack`）沿自己的整棵樹給。
- Client：G 鍵送手上那件的 `Drop`（拳頭不送，不預測）。Sim World 換掉時把還沒收到結果的請求交給 `ClientExchange`；下一個 Sim World 等自己的玩家出現、確認是同一場（match id 相同）後照原編號重送。Solo World 直接放進自己的 `inbox`。

### 和宣告不同的地方（實作時的判斷；修訂 2、3、4 已寫進宣告）

- 修訂 2：疊的放法改成一個 holder 一個 holder 來（原寫法會讓口袋還有空位時先補背包裡的疊，和 S11 不一致，也會改商人、倉庫頁兩個既有判定）。
- 修訂 3：
  - 請求與結果經帳本的 `inbox`／`outbox` 跨 Main 與 Fixed，不用 `ItemAsked` 訊息。Match 的 World 掛 rollback，開場檢查 RB-E8（`engine/modules/rollback/src/StateRollbackStrategy.cpp:112-142`）擋「重演的排程裡讀、重演範圍外寫」的訊息；漏斗因為併了 I2 的撿起必須在 FixedUpdate。按鍵本來也是經資源進 Fixed，同一個做法。
  - Kernel 的 System 最多 16 個參數：玩家的四個 Query 合成一個，`MoveItems` 15 個。
  - 拒絕原因的順序寫明；拆疊放到有別的件又不能併的格＝`SlotTaken`；丟下時場地邊界也當牆。
- 修訂 4（設計審查之後）：正在換、兩端的武器同一步都被搬走 → 換到預設武器（原本停在空格）；漏斗裡的 `NoPlayer` 也不記進帳本（和 `AskItemRequests` 一致）。
- 設計審查也抓到一個和宣告不合的實作：地上的件被請求時回 `Gone`，宣告的定義是 `OutOfReach`（不在自己的樹裡）。已改實作、補測試，宣告不動。

### 第 5 步 設計審查之後的修正

設計審查（Opus／high，general-purpose；只看漏斗與周邊）沒有 blocker。照改的：

| # | 指出 | 處理 |
| --- | --- | --- |
| 1 | `Carry` 只認 held 的件，地上的件回 `Gone` | `MoveStep` 帶地上物品的 Query；held、地上、這一步別人新生的件都算「在」→ `OutOfReach`。測試 `[pvp-i4m-ground-out-of-reach]` |
| 2 | 換槍途中起點與目標兩格同一步都被搬走，`ActiveItem` 停在空格 | `LeaveHand` 補這一條（修訂 4）。測試 `[pvp-i4m-change-both-gone]` |
| 3a | 地上物品表第 2 版的壞樣本不足 | 補缺 `drop_distance`、缺 `reach`、`reach`／`drop_distance` 不是數字四例 |
| 3b | 丟下的場地邊界、落在牆盒頂沒有測試 | `[pvp-i4m-drop-bounds]`、`[pvp-i4m-drop-top]`。出貨的場地邊緣有牆，射線先撞到牆，邊界判斷被蓋住（突變 `pvp-i4m-drop-bounds` 第一次存活）；測試把場地的牆拿掉，模擬邊緣沒有牆的場地 |
| 3c | S6′ 沒檢查拳頭的拔槍時間 | `[pvp-i4m-s6-draw]`：漏斗在 PostUpdate 開始換，下一步 `SwitchWeapons` 換成 0，`readyTick`＝開始的 tick＋1＋拳頭的 `drawSeconds` |
| 3d | `AskItemRequests` 的 `userId`→玩家與 `NoPlayer` 沒有從外面測 | 測試 World 在 PreUpdate 寫 `FromPeer<ItemRequest>`：`[pvp-i4m-ask-user]`、`[pvp-i4m-ask-noplayer]`、`[pvp-i4m-noplayer-unkept]` |
| 4 | `NoPlayer` 一條路記帳、一條不記 | 都不記（修訂 4） |

不改、記為已知限制或後續的：

- 3e「同一步兩人搬同一件」：請求只能動自己樹裡的件，別人的件一律 `OutOfReach`（`[pvp-i4m-reach]` 同一步的案例），設計上不會互搶。
- 交接時 match id 晚到，待送的請求可能被清掉（審查的推測，未查證）：Sim World 在 `matchId` 為 0 時留著 `carried`，只在拿到 match id 且不同場時才丟；`matchId` 從有變沒有的路徑未查。
- `DropPlace` 只看一個點（腳前那一點與一條射線），不看物品的大小；`GroundView` 用的高度固定 1；Client 引用 world 的私有標頭。後兩者是既有寫法，留給之後整理。

### 第 5 步 突變沒殺掉的三條（測試補強，不是程式錯）

- `pvp-i4m-no-ledger`（survived）：原測試的後續請求剛好都被延後的指令蓋掉，看不出樹沒更新。補一段：同一步先把 50 個搬進背包、再把 30 個放進 50 個空出的口袋——樹沒更新時 30 個會併進 50 個。
- `pvp-i4m-drop-wall`（wrong_failure）：面向 +z，原本只在 x 的檢查帶標籤；改成 x、z 一起檢查。
- `pvp-i4m-drop-press-repeats`（wrong_failure）：重複的請求在「手上換成拳頭」之後才出現，原本只有拳頭那段的檢查抓到；在手上清空後加一個「一次按鍵一個請求」的檢查。
- `pvp-pickup-holstered-kept`（build_failed）：突變的 replace 還用舊名字，改成新程式的寫法。

## 改判定的檢證

交使用者確認（照第 2 版的五點）。

### A. 地上物品表升版：`InteractionTests`、`RuleLayerTests` 的輸入（宣告修訂 3）

① 守的性質：讀檔把 `reach` 照原值讀進來、壞資料是讀檔錯誤、`rulesDigest` 跟著每個值變。
② 緩的面：沒有（「讀得進」的例子仍檢查 `reach`，另加 `dropDistance`）。
③ 緊的面：第 1 版從「讀得進」變成讀檔錯誤（新的壞資料迴圈 `[pvp-i4m-ground-items-read-drop]`）。
④ 原本的壞資料迴圈 `[pvp-ground-items-read-reach]` 照舊全部讀不進，判定沒動。
⑤ 證據：兩個檔的 diff；本機 `object_fps_pvp.world` 通過；突變 `pvp-rules-digest-no-ground-items` killed。

### B. 守恆測試擴到容器（`PickupTests.cpp` 的 `[pu-conservation]`，宣告第 7.2 節）

① 守的性質：物品不會憑空出現或消失；每件只在一個地方；Client 有 Match 有的、在同一個位置；子彈總數守恆。
② 緩的面：
  - (d)「每件都是點生成的」→ 不是點生成的件，若是疊（拆疊新生的）也算。
  - (b)「格號不超過角色的格數」→ 不超過它 holder 的格數（容器有自己的格）。
  - (f)「Client 的物品數＝Match 的」→ 扣掉別人容器裡的件（宣告 4.6：看不到）。
③ 緊的面：(b) 加「holder 存在」；新增 (g)：不會放進自己、樹不超過 `kMaxCarriedDepth`；(f) 別人容器裡的件必須在 Client 上**不存在**，其餘照舊逐件比位置，Client 的件數必須等於看得到的件數；新增「請求實際做成超過 20 個」。
④ 緩掉的性質由別的判定守：拆疊新生的疊，子彈數由 (c)「現有子彈＋打掉的＝生成的」守（拆疊若憑空多出子彈，(c) 會失敗）；不是疊的件（槍、背包）仍必須是點生成的。(f) 被扣掉的件由「必須不存在」守，不是不檢查。
⑤ 證據：`PickupTests.cpp` 的 diff；本機 `object_fps_pvp.world` 通過；由守恆測試抓的突變 `pu-pickup-ground-kept`（地上的件撿起後還留在地上）、`pvp-i4m-drop-two-steps`（丟下分兩步、中間不在任何地方）killed。

## 驗證（本機 macOS x86_64，`test` preset）

- `ctest -L "cpu|shader" -j4`：298/298 通過（設計審查修正之後）。第一次完整跑時有 4 個逾時（同時有別的會話在建置，load 約 50），單獨重跑都通過，之後 `-j4` 全過。
- 核心 PvP 改前改後（`gyo_object_fps_pvp_core_script`，靜態連結；改前 `3faf31523`，改後為審查修正之後的工作樹）：一般輸出逐位元組相同；`--check` 通過。`--report` 只差在：協議 hash（多了 `ItemRequestResult v1`）、System 名 `PickUpItems`→`MoveItems`、net Module 的三個 one-end-only 項（`DeliverClientMessages:ItemRequest`、`CollectClientMessages:ItemRequest`、`DeliverServerMessages:ItemRequestResult`）。審查修正前後的 `--report` 相同。
- 突變（D184，只跑相關的）：
  - 第一輪 65 條：61 killed；`pvp-i4m-no-ledger` survived、`pvp-i4m-drop-wall` 與 `pvp-i4m-drop-press-repeats` wrong_failure、`pvp-pickup-holstered-kept` build_failed（原因與處理見上）。
  - 修正後重跑那 4 條加審查修正的 7 條新突變（`pvp-i4m-ground-gone`、`change-both-gone`、`noplayer-kept`、`drop-bounds`、`drop-top`、`s6-no-draw`、`ask-user`）：10/11，`pvp-i4m-drop-bounds` 存活（場地邊緣的牆蓋住了邊界判斷）；補測試後與丟下的另兩條一起重跑 3/3 killed。
  - 合併前的完整重跑另記（背景）。
- 純粹 Code Review 與 L1 三平台：見下一段（跑完補）。
