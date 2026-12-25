<!-- batch: v8-research-interaction-design -->
# 場景物件的互動：按 E 之後發生什麼，由誰決定（`v8-research-interaction-design`）

2026-12-25，研究卡，作者 Opus 5.6／high。上層：主會話（架構師）。只研究，沒有改程式與測試，沒有執行遊戲。

程式的行號照 `origin/master` 的 `3e1312400`，路徑省略 `games/object_fps_pvp/`。標「屍體分支」的照 `claude/pvp-corpse-open` 的 `7be71f1a2`（還沒合併）。

## 0. 摘要

### 0.1 結論

使用者 2026-12-25 在這張卡說：

> 我個人想法是，按鍵E是一個觸發事件，在選定目標後按下E，就會觸發目標的事件，至於會發生什麼和E沒關係，看目標綁定的事件是什麼。你需要的是建立這樣的機制，看下Engine是否有，如果沒有，這個機制是要放在遊戲層，還是放在Engine層。你怎麼看？

**同意，推薦的就是這個設計。機制放遊戲層，Engine 不用改。**

- **Engine 有零件**：Kernel 能把「誰對哪個實體做了什麼」這種訊息送出去，也能讓各種 System 自己讀。
- **Engine 缺一項**：Bevy 可以在單一物件上直接掛「發生這件事就跑這段程式」，我們的 Kernel 沒有。這次用不到，因為綁定是 scene 檔裡的資料，不是程式。
- **不該進 Engine 的**：E 鍵、「被使用」「打開」這些詞、scene 檔裡「這個開關綁那扇門」的寫法。這些是遊戲的規則與內容。
- **遊戲層已經做了一半**：Match 端按 E 只送出「誰對哪個物件按了」，門、箱子各自反應。還缺兩件：Client 端仍然逐一認種類；scene 不能寫綁定。

### 0.2 遊戲裡會是什麼樣子

| 作者想放的東西 | 現在 | 改完之後 |
|---|---|---|
| **冰箱**：能翻找的箱子，只是名字和內容不同 | 用寶箱的資料擺得出來，但標題寫死「宝箱」 | 只寫 scene 資料，程式 0 行 |
| **一種新的能翻找的物件**（資料和寶箱不同） | 除了它自己的程式，還要改 9 處「逐一認種類」的地方 | 只寫它自己的程式 |
| **怪物屍體** | 格子已經照種類；標題固定是「死体」 | 標題從怪物的種類來，畫面不用改 |
| **按了會開門的開關** | 做不到：物件不能指向另一個物件 | 第一個開關要寫一種新物件；門不用改。之後的開關只寫資料 |
| **打開會響警報的箱子** | 做不到 | 箱子不用改；警報器是一種新物件，寫一次。哪個箱子接哪個警報器寫在 scene |

### 0.3 Tab 又打開寶箱，原因不是狀態機

背包畫面的內容是從「Match 記得你上次翻的是誰」推出來的。寶箱翻完之後那份紀錄還留著，所以按 Tab 開背包時，寶箱跟著出現。

修法：Client 自己記「這次開的是誰」。按 E 才有值，Tab 沒有，關掉畫面就清掉。畫面只看這一份。

你擔心的「多一個東西就多一個狀態」，要分兩種看：

- **能翻找的物件**：沒有多。寶箱、屍體、地上的背包共用同一個「背包畫面」狀態。變多的是散在各處的「如果是寶箱…如果是屍體…」。
- **有自己畫面的物件**：確實多了。商人帶來「對話」「商店」兩個，倉庫帶來一個。任務白板也會（見 Q1）。

### 0.4 哪些放物件身上

- **放物件**：能不能互動、伸手多遠、有哪些格子、裡面有什麼、叫什麼名字、按 E 與發生某事時觸發什麼。內容物現在就在物件上，缺的是名字、格子與綁定。
- **不能放物件**：誰正在翻、各自翻出了什麼。例：小林和小王同時翻同一個冰箱，小林已看到 3 件，小王才看到 1 件。放在冰箱上就得在冰箱裡替每個人各記一份，還要保證不把小林看到的送給小王。

### 0.5 已決定的

使用者 2026-12-25 在這張卡回答，原話：「照建議，新畫面加狀態，綁定機制接在前三批後做」。**Q1-A、Q2-A。** 下面保留當時比過的選項。

#### Q1 新增一張「全新的畫面」時，還要不要在狀態機多一個值？

- **背景**：冰箱、怪物屍體這類物件，照推薦的設計不會多任何狀態。剩下的是第 3 輪的任務白板：它有自己的版面和操作。現在遊戲畫面有 9 個狀態，其中對話、商店、倉庫、背包 4 個是「由玩家打開的畫面」。
- **A（建議）←選**：保留。一張全新的畫面加一個值，改 `src/client/Pages.hpp` 一個檔約 3 行。
  - 好處：進入、離開、同時只開一張，都由現成的機制保證。
  - 代價：每多一張全新的畫面，就多一個狀態。
- **B**：4 個合成一個「開著畫面」，另用一份資料記是哪一張。
  - 好處：之後加畫面不碰狀態機。
  - 代價：現有 4 張都要改寫，估約 400 行；進入與離開、從對話換到商店，要自己再寫一次，等於另做一個小狀態機。
- **理由**：B 省下的是每張畫面 3 行，換來的是重做現成的機制。你原話是希望不用狀態機，所以列出來由你選。

#### Q2 「物件綁定事件」什麼時候做？

- **背景**：修 Tab、讓冰箱變成純資料，都不需要它。需要它的是開關、警報、解謎。現在的地圖沒有這些；解謎排在第 3 輪，還沒研究。
- **A（建議）←選**：接在前三批之後就做，第一個內容是「一個開關控制一扇門」。
  - 好處：規則在內容變多之前定下來，任務白板與解謎的研究可以直接拿來用。
  - 代價：估約 1,800 行，會擠到同一時間的其他遊戲功能；第一版的事件種類很少，解謎時多半還要再加。
- **B**：等解謎研究時一起定。
  - 好處：看得到真正的謎題再定，不會漏。
  - 代價：在那之前，開關、警報做不出來；有人先需要時容易寫成一次性的特例。
- **理由**：使用者這次描述的就是這個機制，而且開關與門已足夠驗證它。

---

## 1. 前提

| 前提 | 誰定的 |
|---|---|
| Tab 永遠只開自己的背包；E 才開對象；關頁就忘掉對象；頁面開著時版面不變；沒翻完就關或走遠，全部重來 | 使用者，已定，不重開 |
| 按 E 是對目標觸發事件；會發生什麼由目標決定 | 使用者 2026-12-25（第 0.1 節原話） |
| 全新的畫面在狀態機加一個值（Q1-A）；綁定機制接在前三批之後做（Q2-A） | 使用者 2026-12-25（第 0.5 節原話） |
| Match 用同一步的視線自己找目標；輸入只送「按了 E」 | `../interact-door-declaration.zh-Hant.md` 第 0.1 節 |
| 種類與提示不放進互動的骨架；提示由 Client 端各種類給 | 同上，第 1.1、2.1 節 |
| 兩個人可以同時翻同一個目標 | 屍體分支宣告第 1.4 節 |
| Engine 只給機構；規則由作者選；產品的詞不進 Engine | AGENTS §1 第 1、6 條 |

這份要解決的問題裡，**沒有一件只有 Engine 做得到**（第 6 節）。

## 2. 現況

### 2.1 Match 端：按 E 已經不認種類

```
玩家按 E
└─ JudgeInteractions（src/world/Interaction.cpp:49-64）用視線找目標，送出 Interacted{actor, target, tick}
   ├─ OperateDoors      src/world/Doors.cpp:76-100       目標有 DoorState 才動
   ├─ CountDepartures   src/world/Fixtures.cpp:219-262   目標有 DeployGate 才動
   ├─ JudgeRounds       src/world/RoundEnd.cpp:41-61     目標有 ExtractPoint 才動
   └─ Interact          src/world/MoveItems.cpp:198-226  目標能翻找或能撿才動
```

`include/object_fps_pvp/world/Interaction.hpp:3-9` 的檔頭寫明骨架不認種類、不認提示。這一段就是使用者描述的形狀，只差「綁定」寫死在程式：門一定是開關，箱子一定是翻找。

### 2.2 Client 端：同一次按 E，逐一認種類

| 物件 | 提示 | 按 E 之後的畫面 |
|---|---|---|
| 門 | `PromptDoors` `src/client/InteractionView.cpp:86-98` | 無 |
| 地上的物品、背包 | `PromptPickups` `src/client/GroundView.cpp:31-46` | 屍體分支：`InventoryScreen.cpp:541` |
| 屍體 | `PromptCorpses` `src/client/CorpseView.cpp:21-31` | 屍體分支：`InventoryScreen.cpp:542` |
| 寶箱 | `PromptChests` `src/client/FixtureView.cpp:84-87` | `OpenInventory` `src/client/InventoryScreen.cpp:533` |
| 倉庫 | `PromptStash` `FixtureView.cpp:70-73` | `OpenStash` `src/client/ClientWorld.cpp:2358-2362` |
| 商人 | `PromptMerchants` `FixtureView.cpp:63-66` | `OpenTalk` `ClientWorld.cpp:2257-2264` |
| 出擊 | `PromptDeploy` `FixtureView.cpp:41-50` | 無；`InventoryScreen.cpp:531` 另外記「問過要離開」 |
| 撤離 | `PromptExtract` `FixtureView.cpp:77-80` | 同上 |

固定物件另有一個 enum：`FixtureKind { Merchant, Stash, Deploy, Extract, Chest }`（`src/client/ClientExchange.hpp:109`），由 `FixturesOf` 逐種收集（`FixtureView.cpp:109-119`）。

### 2.3 畫面的內容從別處推出來

`InventoryOf`（`src/client/InventoryScreen.cpp:97-149`）排出背包畫面要顯示的東西：

1. `:127-130` 讀自己玩家的 `Searching`，`holder` 不是 0 就當作「開著那一個」。
2. `:137-138` 再問它是屍體還是寶箱，記成兩個 bool。
3. `src/client/InventoryView.cpp:258` 用這兩個 bool 選標題與版面。

`Searching` 是 Match 的「正在翻誰、下一件何時出現」。全部翻完之後 `holder` 不清（`src/world/Search.cpp:126-138` 只在死亡、走遠、目標被撿走或不能翻時清）。它也不能一翻完就清：從箱子拖東西出來時，Match 用它判斷「你能不能從那裡拿」（`src/world/MoveItems.cpp:142`）。所以站在箱子旁按 Tab，`InventoryOf` 仍然排出箱子。

屍體分支修了一半：`StopUnseenSearch`（`ClientWorld.cpp:2648-2659`）在沒有畫面時把翻找蓋掉，但 `:2649` 只管「還有東西沒翻完」的。**翻完的寶箱，按 Tab 仍會跟著出現。** 這是讀程式推得，沒有執行確認。分支的宣告（`7be71f1a2`）也已記下這件事，並寫明使用者決定先研究再改，不在那一版改。

同一份宣告第 1.4、1.5 節列了兩個相關的限制：等回覆時按 Tab，回覆到了版面會換；翻完過的目標正在翻新放進去的東西時按 Tab，版面會換一次。原因相同。

### 2.4 現在多加一種「站著、能翻找」的物件，要改的地方

| # | 位置 | 內容 |
|---|---|---|
| 1 | `include/object_fps_pvp/world/Fixtures.hpp:82-92` | component 與宣告 |
| 2 | `src/world/Fixtures.cpp:46`、`:174-188` | hash、讀 scene |
| 3 | `src/world/Fixtures.cpp:320-327` | 登記成一種 scene 物件 |
| 4 | `src/world/SceneKinds.cpp:11-12` | 種類表加一項 |
| 5 | `include/object_fps_pvp/world/ItemTree.hpp:62-66` | `StandingSlots` 多一個 `if` |
| 6 | `ItemTree.hpp:69-81` | `StandingHolders` 多一個 Query 與分支 |
| 7 | `src/world/LootChests.cpp:42-53` | 內容怎麼放進去；另有它的登記、`CMakeLists.txt`、戰利品來源的列舉 |
| 8 | `src/client/ClientExchange.hpp:109` | `FixtureKind` 多一個值 |
| 9 | `src/client/FixtureView.cpp:84-87`、`:156` | 提示的 System 與登記 |
| 10 | `FixtureView.cpp:116` | 收集 |
| 11 | `src/client/InventoryScreen.cpp:533` | 按 E 開背包畫面的條件 |
| 12 | `InventoryScreen.cpp:137-138`、`include/object_fps_pvp/client/InventoryView.hpp:76-77` | 多一個 bool |
| 13 | `src/client/InventoryView.cpp:258` | 選標題 |
| 14 | `assets/object_fps_pvp/ui/pvp_inventory.json:526-531`、`:889-893`、`:1026-1030` | 值的清單與左右標題 |

1～3、7 是新種類自己的東西，本來就要寫。4 是登記表。**5、6、8～14 這 9 處是中央在認種類**，是要拿掉的。只想換標題的冰箱不用走這條路，在寶箱資料加一個選填的 `name` 就夠。

佐證：寶箱實際加進來的兩個 commit 是 `d94693542`（18 檔，+249／−40）與 `8e99cf7fc`（11 檔，+307／−74）；整個 PR #615 含測試與突變清單是 51 檔，+1448／−300。

### 2.5 已經做對的，不用動

- **內容物在物件側**：物品帶 `ItemIn{holder, slot}`，Kernel 維護反向的 `HeldItems`。
- **寶箱打錯會在載入時報錯**：`Fixtures.cpp:174-188` 檢查戰利品表存在、件數不超過格數；`Scene.cpp` 的錯誤帶第幾個物件與 id。
- **沒翻出的東西不送**：`src/world/PvpWorld.cpp:1742` 起的 `ShowPlayers` 問的是「持有者是不是玩家」，不是問哪一種。新種類漏了什麼，只會少顯示，不會洩漏。
- **兩端都有 scene 物件**：Client 自己讀同一份 scene，用 `sceneDigest` 比對。所以 Client 不必等 Match 告訴它「這是什麼」。

## 3. 別人的做法

查證等級：**原始碼**（本機 `~/Code/GitHome`，附行號）、**官方文件**、**第三方文件**。

### 3.1 對照

| 家 | 物件怎麼說明自己 | 觸發之後 | 綁定寫在哪 | 打錯時 | 查證 |
|---|---|---|---|---|---|
| **Bevy** `6a911653f` | 實體帶 component；也能在單一實體掛 observer：`.spawn(Mine).observe(explode_mine)`（`examples/ecs/observers.rs:116-121`） | `Explode{entity}` 先跑全域的，再跑掛在該實體的（`crates/bevy_ecs/src/event/trigger.rs:206-240`） | 程式 | 編譯期 | 原始碼 |
| **Godot** `94fc09c` | 節點的 script 宣告 signal | `emit_signalp` 當場逐一呼叫連線的函式（`core/object/object.cpp:1256`） | 場景檔的 `[connection]` | 節點不存在就跳過、不報（`scene/resources/packed_scene.cpp:745-752`）；函式名錯要到觸發時才知道 | 原始碼 |
| **Source** 2013 | 每種類別宣告輸出與輸入：`DEFINE_OUTPUT`、`DEFINE_INPUTFUNC`（`src/game/server/ai_basenpc.cpp:10727-10768`） | `m_OnDeath.FireOutput(…)`（`:517`）；收的一方 `AcceptInput(名字, …)`（`:8196-8201`） | 地圖檔：輸出、目標名、輸入、參數、延遲、是否只發一次 | 編輯器把不存在的目標標紅[^valve]；執行時的行為未確認 | 原始碼（部分檔）＋第三方文件 |
| **DOOM 3** `a9c49da5` | 每個實體有 `targets` 清單 | 只有一種事件「activate」，收的一方自己解釋（`neo/game/ai/AI.cpp:3358-3359`、`:4900-4903`） | 地圖檔 | 未確認 | 原始碼（部分檔） |
| **Lyra** | 物件實作 `IInteractableTarget`，交出選項清單 | 選項帶「給玩家的能力」或「在物件上執行的能力」；按鍵只負責觸發 | 程式與 Blueprint | 未確認 | 官方[^lyra]與第三方文件[^x157] |

另外兩點：

- **flecs** 的手冊建議能用 system 解的就用 system，observer 留給低頻與結構變化（`docs/ObserversManual.md:106-126`，本機文件）。
- **MassSample** 的 SmartObjects 是獨占式：先佔住物件再互動（`README.md:1180`）。GYO 已定兩人可以同時翻，不採用。

### 3.2 共同點，與要避開的

共同點：

1. **發出事件的一方不知道會發生什麼，由收的一方決定。** 五家都是。直接談「按鍵互動」的，這次只有 Lyra（文件），做法和使用者的想法一致；其他四家引的是死亡、爆炸這類事件，形狀相同。既有研究第 1.5 節另外比過四家的按鍵互動，結論也一樣。
2. **有關卡編輯的三家（Source、DOOM 3、Godot）都把「誰接誰」放在地圖或場景檔**，不寫在程式裡。
3. **既有研究查過的四家，都沒有把「可互動」放進引擎核心**（`../interaction-dialogue-research.zh-Hant.md` 第 1.5、1.6 節）。

要避開的：

- **Godot 靜默跳過接錯的連線。** GYO 的 scene 讀檔本來就能指出第幾個物件錯，照這個標準。
- **Godot 當場遞迴呼叫。** 原始碼在觸發前先斷開只發一次的連線，註解寫明是防遞迴（`object.cpp:1301`）。Bevy 的巢狀觸發也是一口氣跑到沒有為止（`crates/bevy_ecs/src/observer/distributed_storage.rs:123-125`）。
- **Source 同一時刻的事件先後不保證**，第三方文件建議自己加小延遲[^srcents]。GYO 的 Match 要每次結果相同，不能這樣。

## 4. 候選

### 4.1 五個候選

| | 做法 | 用「開關開門」說明 |
|---|---|---|
| **C1 能力 component** | 物件帶「我能做什麼」的資料，通用的 System 讀它 | 開關帶 `Opens{門}`，有一個 System 專門讀 |
| **C2 選項清單**（Lyra） | 物件回答「對著我可以做哪些事」，畫面照清單顯示 | 開關回答：提示「押す」 |
| **C3 事件綁定**（Source） | 物件宣告會發出什麼、能接受什麼；scene 把兩邊接起來 | scene 寫「901 被使用 → 1 號門 toggle」 |
| **C4 推送式事件**（Kernel 的 `Trigger`＋`Observer`） | 對目標觸發事件，各種類的 observer 反應 | 按 E 觸發 `Used`，開關的 observer 再觸發門的 `Toggle` |
| **C5 登記表**（Command／Strategy） | 一張「種類 → 函式」的表 | 表裡登記開關的函式 |

### 4.2 新增四種東西要改什麼

| | 冰箱 | 怪物屍體 | 開關 | 響警報的箱子 |
|---|---|---|---|---|
| **C1** | 資料 | 生成時多放 component | 新 component＋System，而且要認識門 | 箱子要多一個認識警報的 component |
| **C2** | 資料 | 生成時多放名字 | 解決提示，不解決「按了之後」 | 不解決 |
| **C3** | 只有它解決不了格子與標題 | 同左 | 新物件一種；門不改 | 警報器一種；箱子不改 |
| **C4** | 同 C3 | 同 C3 | 開關的 observer 要知道是哪扇門，仍要一份綁定資料 | 同左 |
| **C5** | 表加一列 | 表加一列 | 表加一列，函式裡要認識門 | 要改箱子的函式 |

沒有一個候選單獨夠用。C1 解決「是什麼、裝什麼」，C2 解決「畫面顯示什麼」，C3 解決「觸發什麼」。

### 4.3 權威、錯誤、連鎖、畫面

| | 權威與預測 | 作者寫錯 | 連鎖與先後 | 畫面 |
|---|---|---|---|---|
| **C1** | 效果在 Match；Client 從 scene 就有同一份 component | 讀 scene 時檢查 | 沒有連鎖 | 只解決容器這一張 |
| **C2** | Client 自己算提示與要開的畫面；Match 仍自己判 | 編譯期 | 沒有連鎖 | 一個 System 處理全部種類 |
| **C3** | 只在 Match 跑，結果照現有的方式複製（門的 `DoorState`） | 讀 scene 時檢查目標、事件、動作都存在 | 一步傳一段，先後固定（第 5.4 節） | 不處理 |
| **C4** | 可行，但翻找、撤離要多繞一層 | 同 C3 | 一次觸發跑到底；環會停不下來 | 不處理 |
| **C5** | 同 C1 | 表的鍵錯，讀檔時檢查 | 函式互相呼叫，要自己防環 | 表裡再放一欄 |

**C4 為什麼不選。** 概念和使用者說的最像。用 Kernel 的 `Message` 帶上目標，表達的是同一件事，現有的 `Interacted` 就是這樣。差別在三點：

1. **綁定還是要另外存。** Kernel 的 observer 是全域的，不能掛在單一實體上（`docs/architecture/target/kernel.zh-Hant.md` RC 32 記了何時該提出來）。這裡偏離 Bevy 的 `.observe()`，理由是：綁定由 scene 的作者寫，本來就要是資料；掛程式解決不了「901 號接 1 號」。
2. **一次觸發會跑到底。** 接成一圈時停不下來；`Message` 可以一步只傳一段（第 5.4 節）。
3. **多繞一層。** 權威的檢查 AU-E6 不讓 observer 直接寫「不回滾的判定資料」（`engine/modules/authority/src/ServerAuthorityStrategy.cpp:196-206`），翻找、撤離的紀錄都是這種。observer 可以再送 `Message` 給 System 去寫，但那就等於直接用 `Message`。

**C5 為什麼不選。** System 的資料存取從參數推出（同檔 DI-KS 1）。一個 System 呼叫表裡所有種類的函式，就得宣告全部種類的讀寫；每加一種都要改它的參數，又回到中央認種類。

### 4.4 推薦：C1＋C2＋C3 各取最小的一份

- C1 只取**容器**：格子與名字。
- C2 只取**一個物件一個選項**。同一個物件兩種操作（門：開／上鎖）沒有人要，不做。
- C3 不取延遲、參數、只發一次，等有內容需要再加。

## 5. 推薦的設計

名稱是暫定的，動工的宣告再定。

### 5.1 整體

```
Match（決定發生什麼）
  按一下 E ► used ─┐
  按住 E ──► held ─┤
                  ├─► RunBindings ──► Act{actor, target, action} ─► 門 toggle／open／close
  物件發生了事 ────┘    查物件身上的綁定                             ├► 容器 search
        ▲                                                       ├► 地上物品 pick_up
        │                                                       └► 出擊 deploy、撤離 extract
        └──── 效果的 System 送出（下一步才處理）◄────────────────────┘

Client（決定顯示什麼，讀同一份綁定）
  看著物件 ─► 查它的 used 綁到誰的哪個動作 ─► 那個動作的樣子 ─► 提示
  按 E ───► 同一個動作要開畫面 ─► 記下「這次開的是誰」──────► 畫面
```

**兩端都從綁定出發。** Client 的提示與畫面跟著「綁到的動作」走，不跟著「物件是哪一種」走。否則把寶箱的 `used` 換成響警報之後，Match 只響警報，Client 卻還顯示「調べる」並等一個不會來的回覆。

### 5.2 放在物件身上的

```cpp
// 能翻找的東西有哪些格子。寶箱、冰箱、屍體都帶這一個；StandingSlots 只讀它。
struct Container { ContainerSlots slots; };   // 編號的 n 格，或某個角色種類的格子

// 標題。只給畫面用，不進 sceneDigest，所以和 Container 分開。
struct DisplayName { std::string text; };

// 發生什麼事時，對誰做什麼。
struct Bindings { std::vector<Binding> list; };   // {event, target, action}
```

- **`ContainerSlots` 分兩種，但分的不是物件種類**，是「格子怎麼排」：一排編號格，或照身體部位。冰箱是前者，怪物屍體是後者。現在用 `inventory.corpse` 選版面的地方，改問這個。
- **地上的背包維持現在的路**：格子來自物品定義。能不能翻找仍有兩個來源：「有 `Container`」或「地上的物品而且是容器」，不會隨物件種類增加。

**誰放上去：** 誰生成這個實體，誰放。

| 實體 | 誰放 `Bindings` | 預設 |
|---|---|---|
| 門 | scene 的種類 | `used` → 自己 `toggle` |
| 寶箱 | 同上 | `used` → 自己 `search` |
| 出擊、撤離 | 同上 | `used` → 自己 `deploy`、`extract` |
| 商人、倉庫 | 同上 | `used` → 自己 `talk`、`open_stash`（只有 Client 有反應，Match 不做事） |
| 屍體 | `PoseCorpses`（`src/world/Corpses.cpp:144-159`，兩端都跑，現在就在這裡放 `Interactable`） | `used` → 自己 `search` |
| 地上的槍、彈藥 | `PoseGroundItems`（`src/world/GroundItems.cpp:34-48`） | `used` → 自己 `pick_up` |
| 地上的背包 | 同上 | `used` → 自己 `search`；`held` → 自己 `pick_up` |

屍體的 `Container` 與 `DisplayName` 由兩端各自從 `Corpse::character` 推出，名字寫在角色資料，**連線內容不變**。

### 5.3 綁定

**scene 沒寫就用預設，寫了就取代。** 現有的 scene 檔不必改，行為不變。

scene 檔的寫法（草案，放在物件的外層，因為每一種都能用）：

```json
{ "id": 901, "set": "switches", "data": { "at": [3, 0, 2] },
  "on": { "used": [ { "target": 1, "action": "toggle" } ] } }

{ "id": 1, "set": "doors", "data": { "hinge": [14, 0, 4] },
  "on": { "used": [] } }

{ "id": 810, "set": "chests", "data": { "slots": 8, "table": "fridge", "name": "冷蔵庫" },
  "on": { "opened": [ { "target": 951, "action": "start" } ] } }
```

- 第 1 個：按開關，切換 1 號門。提示用門 `toggle` 的樣子，也就是「開ける」或「閉める」。
- 第 2 個：手推不開的門。`used` 寫成空的，按 E 沒有反應，也不顯示提示；開關仍然打得開。門的程式不用改。
- 第 3 個：打開就響的冰箱。沒有寫 `used`，所以按 E 照預設翻找。`opened` 的意思是「有人按 E 打開它」，翻完之後再打開也算一次。

**名字由種類自己宣告。** 每一種多兩份清單：會發出的事件、能接受的動作。沒有中央的 enum。讀檔時換成編號，執行時不比字串。

**讀 scene 時檢查，錯了就不載入：**

| 作者寫錯 | 訊息的樣子 |
|---|---|
| `"target": 99`，沒有 99 號 | `object 3 (id 901): on.used[0]: no object 99` |
| 對門寫 `"action": "opne"` | `…: 'doors' has no action 'opne'` |
| 對門寫 `"on": {"opened_by": …}` | `…: 'doors' has no event 'opened_by'` |
| 一個 `used` 綁了兩個會開畫面的動作 | `…: only one action of 'used' may open a page` |

- 要讀完全部物件才能檢查，所以是現有讀取之後的第二遍。
- **綁定要進 `sceneDigest`**。`SceneDigest`（`src/world/Scene.cpp:66-80`）現在只收 id、種類與 `data`，外層的 `on` 不會自動進去；漏了的話，兩端綁定不同也連得上。標籤從 `scene/2` 改成 `scene/3`。
- **格式版本維持 1。** `docs/scene-format.zh-Hant.md` 第 6 節規定加必填欄位或改意思才加一，`on` 是選填。同時把物件外層認不得的欄位改成報錯，現在會被靜默忽略。

### 5.4 執行順序、連鎖與迴圈

- **按 E 的效果和現在同一步**：`JudgeInteractions` → `RunBindings` → 各效果。`MoveItems` 對同一個玩家仍照「按 E → 按住撿起 → 畫面上的請求」的順序（`src/world/MoveItems.cpp:290-297`）。
- **效果引發的事件，下一步才處理。** 例：按開關（第 1 步）→ 門開，門送出事件 → 警報開始（第 2 步）。Kernel 的 `Message` 在容量內不漏讀、可以跨步（`kernel.zh-Hant.md` DI-KS 10）；滿了會丟最舊的一筆並留下紀錄。
- **接成一圈不會卡死，也不會越滾越多**：每一步只傳一段；同一步裡「同一人、同一目標、同一動作」只算一次。所以一步的量有上限，看得到的是兩扇門一直動。不在讀檔時擋：互相接的兩個開關是合法的內容。
- **每次結果相同**：玩家照 id 升冪、同一物件的綁定照檔案順序、訊息照寫入順序。不使用延遲。
- **觸發的人可能已經死了，或沒有這個人。** 連鎖晚一步，計時器也沒有人。需要人的動作（`search`、`pick_up`、`deploy`、`extract`）自己檢查：沒有人或已死亡就不做。撤離現在靠按 E 那一步的檢查（`src/world/RoundEnd.cpp:49-52` 自己不查），要補上。
- **回滾**：這些 System 只在 Match 與單機跑，照現有寫法宣告重跑時跳過。寫者與讀者都在固定步裡，符合 RB-E8（`engine/modules/rollback/src/StateRollbackStrategy.cpp:112-143`）。
- **兩人同一步按同一個開關**：各算一次，`toggle` 會切兩次、等於沒動，和現在兩人同時按門一樣。要避免就綁 `open` 或 `close`。
- **除錯**：`Act` 是一筆一筆的資料，帶誰、從哪個物件、對哪個物件、做什麼；scene 的 id 就寫在檔案裡，對得回去。

### 5.5 Client：一個提示、一個開畫面

每一種物件的 Client 程式，把自己每個動作的樣子寫成目標身上的 component（畫面用的那個 World）：

```cpp
struct ActionFace {
    ActionId action;
    std::string prompt;              // 已填好參數的提示；門照現在開或關決定
    std::vector<std::string> info;   // 附加行，例如地上物品的名稱與數量
    Opens opens;                     // 不開畫面、容器、商人的對話、倉庫
    bool leaves;                     // 出擊、撤離：等 Match 回覆前，Tab 不開背包
};
```

- 提示 System 只有一個：焦點 → 綁定 → 目標的 `ActionFace`。開畫面的 System 也只有一個。8 個提示與開畫面的分支（第 2.2 節）收成這兩個，`FixtureKind` 拿掉。
- 各種類由自己的 System 寫自己的 `ActionFace`，不是一張函式表，所以沒有 C5 的問題。門現在放在 `ClientDoors` 這份 Resource（`src/client/InteractionView.cpp:86-98`），要改成實體上的 component。
- `Opens` 的值是**畫面**的種類，不是物件的種類。冰箱、屍體、寶箱都是「容器」。
- **怎麼知道開哪一頁**：Client 有同一份綁定，自己就知道，連線內容不用加。容器仍照已定的規則，等 Match 回覆「正在搜這一個」才開；對話與倉庫不經 Match，當下就開。
- 按鍵綁成空的，就不顯示提示。沒有提示文字的動作（警報 `start`）用一句通用的「使う」。

### 5.6 「這次開的是誰」

Client 的一份資料：`Opened{target}`，放在畫面用的那個 World。

| 時機 | 值 |
|---|---|
| 按 E，動作要開容器 | 那個容器 |
| 按 Tab | 0 |
| 關掉畫面，不管怎麼關 | 0 |
| 按 E 之後、背包畫面打開之前，離開了遊戲畫面（開選單等） | 0 |

- **顯示**：背包畫面只在 `Searching.holder` 等於 `Opened.target` 時排出右邊的目標。這一步在畫面用的 World 排版時做；打開畫面的條件看的是沒有過濾的 `Searching`。
- **停止翻找**：屍體分支的 `StopUnseenSearch` 改成「還有東西沒翻完，而且正在翻的不是這次開的，就要求停止」。「沒翻完」這個條件要留著：翻完的目標 Match 不理會停止，拿掉會一直重複要求。
- 它取代分支的 `searchAsked`。注意分支的 `ForgetSearchAsked` 在進入背包畫面時也會跑，不能照搬，否則剛記下的對象會被清掉。

第 2.3 節的三個現象都是「顯示的東西不是這次開的」，用同一條規則擋掉。

**比過的另一個做法：關頁時讓 Match 也忘掉。** 只做這個不夠：

- 等 Match 回覆的那段時間按 Tab，仍會看到舊的。
- 翻完的箱子再打開，要多等一個網路來回，現在是立刻。
- 拖出東西後馬上關畫面，若請求在路上遺失、晚一點才到，會被拒絕（`MoveItems.cpp:142`）。現在只有「還沒翻完」的才有這個限制。

所以 Match 的紀錄維持現狀，由 Client 決定顯示什麼。

### 5.7 屬於物件，還是屬於玩家與物件之間

| 資料 | 放哪 | 理由 |
|---|---|---|
| 能不能互動、伸手多遠、格子、名字、綁定 | 物件 | 誰來看都一樣 |
| 內容物 | 物件（`ItemIn`，已經是） | 小林拿走一件，小王也少一件 |
| 門開著沒有、箱子補過沒有 | 物件（已經是） | 全場只有一個答案 |
| 正在翻誰、翻到第幾件（`Searching`） | 玩家 | 兩人進度不同；死亡、走遠時跟著玩家清掉 |
| 翻出了什麼（`Revealed`） | 玩家 | 每人不同；而且不能讓別人知道 |
| 這次開的是誰（`Opened`） | Client 自己 | 只影響自己的畫面，Match 不需要知道 |
| 正在看哪個（焦點） | Client 自己；Match 另外自己判 | 同上 |

使用者說「不應該放在人身上而是應該放在場景物件身上」，括號裡列的三項（能不能調查、內容物、觸發什麼）全部在物件側。留在玩家側的只有「進度」與「開著誰」。

## 6. Engine 有沒有、該放哪

| 需要的 | Engine 有沒有 | 放哪 | 理由 |
|---|---|---|---|
| 送「對哪個目標發生了什麼」 | 有：`Message`（`engine/ecs/kernel/include/engine/kernel/Params.hpp:522`、`:554`） | 直接用 | |
| 找看著誰 | 有：射線 | 直接用，已在用 | |
| 對目標推送、沿父子往上傳 | 有：`Commands::Trigger`、`On<E>`（`Params.hpp:627`、`:1528`） | 不用 | 第 4.3 節的兩個衝突 |
| 掛在單一實體上的 observer | **沒有**；Bevy 有（`.observe()`） | 這次不提 | 綁定是 scene 資料，不是程式裡的掛載。RC 32 寫的提出條件（量到熱點，或每個 observer 都得先篩目標）也沒有到 |
| E 鍵、「被使用」、提示 | 沒有 | 遊戲層 | 規則與產品的詞（AGENTS §1 第 1、6 條） |
| 綁定：事件 → 目標 → 動作 | 沒有 | **遊戲層** | 見下 |

**綁定機制本身不含產品的詞，為什麼不放 Engine？**

- 只有一個使用者。它靠 scene 檔的物件 id 與種類表，這兩樣都是 `object_fps_pvp` 自己的資料契約，Engine 裡沒有。搬綁定就得連 scene 格式一起搬。
- 遊戲層做得到，不需要 Engine 開任何口。
- 對照：Bevy 給的是觸發的機制，綁定寫在遊戲程式。Godot 與 Source 把綁定放在引擎側，因為場景格式與編輯器也是它們的。
- **移到 Engine 的觸發條件**：第二個產品要用同一種綁定，或場景編輯器變成兩個產品共用。為此寫的時候，`RunBindings` 與讀檔檢查放在自己的檔，不認任何種類，搬的時候不用拆。

**機制缺口：一項，不擋這個設計。** 就是上表「掛在單一實體上的 observer」。

## 7. 拆批

行數含測試與突變清單，是估計。參考：寶箱第 2 個 PR（#615）實際 +1448／−300；屍體分支的測試與突變清單實際是估計的 1.5～1.9 倍（該宣告第 6 節）。

| 批 | 內容 | 估計 | 前置 |
|---|---|---|---|
| **第 1 批** | `Opened`：Tab 不帶對象、關頁就忘、版面不變（第 5.6 節） | 約 250 | `v8-product-pvp-corpse-open` 合併 |
| **第 2 批** | `Container`、`DisplayName`：`StandingSlots` 只讀它；寶箱多一個 `name`；拿掉 `corpse`、`chest` 兩個 bool | 約 700 | 第 1 批 |
| **第 3 批** | `ActionFace`：提示與開畫面各收成一個 System；拿掉 `FixtureKind` | 約 1,000 | 第 2 批 |
| **第 4 批** | 綁定：`on`、`RunBindings`、`Act`；一種開關 | 約 1,800 | 第 3 批（Q2-A） |

每一批合併後都成立：第 1 批修好使用者看到的問題；第 2 批之後冰箱是純資料；第 3 批看起來不變；第 4 批才有開關。第 3 批時綁定還不存在，`used` 固定是自己的預設動作；第 4 批才插入查綁定這一段。

**第 1 批要不要併進屍體分支？建議不併，接在它後面單獨出一個小 PR。**

- 內容上最適合併：它改的就是那條分支新寫的 `searchAsked`、`StopUnseenSearch`、`OpenInventory`。
- 但使用者已決定那一版不改（分支宣告 `7be71f1a2`），那張卡的範圍也已凍結在 2,650 行。不含文件，分支對 master 現在是 +2,508／−383，只算新增也只剩 142 行。
- 晚一個 PR 沒有讓情況變差：同樣的問題在 master 上已經有了（#615）。

其餘三批都另開。

**先後的建議**：第 2 批排在怪物掉落（M4）與背包小視窗之前。兩者都會碰容器的格子；怪物屍體的標題也要用第 2 批。

模型／檔位建議：四批都是 Opus／high。第 4 批動 scene 資料格式，是上段。

## 8. 後面的功能撐不撐得住

| 功能 | 結果 |
|---|---|
| **怪物掉落（M4）** | 撐得住。怪物死後是同一種屍體實體（`monster-ai-research.zh-Hant.md` 第 6 節），帶自己種類的格子與名字。屍體只有預設的綁定，作者改不了；要做「殺了 Boss 門就開」，得讓生成點帶綁定，加在第 4 批之後 |
| **任務白板** | 撐得住。新的一種 scene 物件，它的動作指向新的一張畫面。照安全屋研究第 5.2 節不經 Match。狀態多一個（Q1） |
| **解謎** | 部分。單純的「按了就開」夠用。「三個開關都按了才開」需要一種會記數的物件：它接受動作、數到了就發出事件。形狀不用改，是一種新物件。密碼鎖要把輸入的內容送給 Match，是另一個題目，留給解謎研究 |
| **背包小視窗** | 撐得住。「小視窗開著哪個背包」和 `Opened` 是同一類資料，都是 Client 自己的，不是狀態。它的「沒背著的背包有格子」走物品定義，不走 `Container`，兩者不衝突 |
| **#429 的門** | 撐得住但用不到多少。穿過去是「走進」不是按 E，傳送本身也不是綁定的動作。能用到的是第一段：開門、關門走同一個 `Act`。要有「走進某個範圍」的事件時，加一種會發出 `entered` 的物件 |

## 9. 我自己判的（可以推翻）

- **J1**（使用者 2026-12-25 決定，原話「J1 照預設，通知主會話」）：畫面開著時目標不見了（地上的背包被別人整個拿走、被帶離範圍），就關掉畫面。理由：已定「頁面開著時版面不變」。這會取代屍體分支宣告第 1.5 節「走遠：不會關，換成只有自己的版面」那一列。要等 Match 處理過那次 E 之後才判，否則走出範圍又馬上回來開同一個箱子時，有延遲會閃一下就關。
- **J2**：第一版只有「按一下」和「按住」兩種，沒有選單讓玩家挑動作。
- **J3**：第一版的綁定沒有延遲、參數、只發一次。警報重複 `start` 時照常響著，不需要「只發一次」。
- **J4**：scene 沒寫 `used` 用預設，寫了就取代，不是附加。這樣才寫得出「手推不開的門」。

- **J5**：敵對式檢查（Opus 5.6／high，2026-12-25）建議在讀檔時警告環、每步設處理上限。沒有採用：同一步去掉重複就有上限，環本身是合法內容。其餘指出的錯誤都已改進本文。

## 10. 沒有確認的

- 沒有執行遊戲。第 2.3 節「翻完的寶箱按 Tab 仍出現」是讀程式的結論，和使用者看到的現象相符。
- 第 5 節的設計只在紙上走過，沒有試做。
- **Source** 的連線怎麼排隊、執行時目標不存在會怎樣、有沒有防迴圈：本機沒有這幾個檔，兩份第三方文件也沒寫。Valve 自己的 wiki 拒絕自動讀取（403），沒有繞過。
- **Lyra** 只讀了文件，沒有讀原始碼。兩份文件都沒說伺服器會不會再驗距離、兩人搶同一個物件怎麼辦。

**想看原始碼時可以下載的**（要先得到使用者同意；大小沒有查）：Source SDK 2013 的 `src/game/server/` 裡 `cbase.cpp`、`entityoutput.h`、`baseentity.cpp`，來源 `github.com/ValveSoftware/source-sdk-2013`。不影響這次的結論：GYO 的連鎖規則由自己的決定性要求決定。

[^valve]: Valve Developer Union，*Entity Interactions in Source's Input/Output System*，<https://valvedev.info/guides/entity-interactions-in-sources-input-output-system/>。
[^srcents]: Source Entities wiki，*IO events*，<https://srcents.miraheze.org/wiki/IO_events>。延遲、只發一次、`!activator` 也在這一頁。
[^lyra]: Epic Games，*Lyra Interaction System*，<https://dev.epicgames.com/documentation/en-us/unreal-engine/lyra-sample-game-interaction-system-in-unreal-engine>。
[^x157]: *LyraStarterGame Interaction System*，<https://x157.github.io/UE5/LyraStarterGame/Interactions/>。
