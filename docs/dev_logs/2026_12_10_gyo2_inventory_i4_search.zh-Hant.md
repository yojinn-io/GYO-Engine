<!-- batch: 2026_12_10_gyo2_inventory_i4_search -->
# 2026-12-10 翻找：E 開始搜、逐件翻出、只給翻出的人看（`v8-arch-gyo2-inventory-i4-search`）

Owner：Object_FPS_PVP（GYO2 主會話開的 I4-search 任務卡）。分支 `claude/gyo2-inventory-i4-search-115668`（開向 `gyo2`，draft PR #475）。模型／檔位：實作 Opus／high（實際 Opus 5.5）。

## 為什麼

背包 I4 統合（`inventory-i4-integration-declaration.zh-Hant.md`）的 S12（翻找與可見性）與 S11 的擴充（從正在搜的 holder 拿、放），以及 N2 的上限值。使用者在本卡定的：Q1＝C（原話「照建議，選 C，操作上實際和B差不多，但是成本卻低了好多。」：E 開始搜，正在搜地上的容器時再按 E 整個撿起，屍體再按 E 不做事）；Q2＝A（原話「選 A，把 Minecraft 對照和 D 一起轉過去」：只有打斷會停，不加 `StopSearch`）；動工核准「核准 #476 #475 動工」（宣告修訂 7，`1abc6c321`）。

## 經過

宣告：[inventory-i4-search-declaration.zh-Hant.md](../architecture/target/v2/inventory-i4-search-declaration.zh-Hant.md)（修訂 7）。

- 第 1～3 步一起做（規則與 component、漏斗、可見性互相依賴：漏斗要 `Revealed` 才判得出 `NotRevealed`，可見性要漏斗放進去的件才測得到）。
- 第 4 步：量測程式與量測。
- 第 4 步之後**停下**：宣告第 9.2 節第 2 條（第 7 節以外的既有測試要改判定才過）。改判定的檢證寫在下面，交使用者確認。使用者確認 B、C（side chat 原話「確認」，主會話轉交，HANDOFF `v8-arch-gyo2-1210-475-judgment-b-c`），進第 5 步。
- 第 5 步：merge gyo2（`964ff4af5`；含 #469、#468）、相關突變、設計審查與純淨 Code Review、照審查改（宣告修訂 8）、L1。

## 做了什麼

### 第 1 步 規則、component、N2

- `rules/search_rules.json`（`{ "version": 1, "seconds": 0.5, "order": "slots" }`）：`sim::SearchRules`、`ParseSearchRules`（`seconds` 有限正數必填；`order` 只認 `"slots"`；多的鍵、別的版本是讀檔錯誤）。共通規則的種類 `search`（兩端必填），進 `rulesDigest`（格式標籤 `rules/11` → `rules/12`）。
- `Searching{holder, next}`、`Revealed{(root, item) 排序}`：每個玩家都有（Query 沒有 optional 項；`holder == 0`＝沒在搜）。權威的 component、`NoRollback`；Match 用私有複製（`privateComponent`），`ShowPlayers` 只對自己的連線 `ShowPrivate`。codec 第 1 版：`Revealed` 的件數先檢查剩下的位元組，讀回來要排序且不重複。
- `match/match.json` 第 2 版，必填 `"replication": { "spawn_bytes_per_tick": 2048 }`（正整數）→ `MatchConfig::spawnBytesPerTick` → `WorldOptions::spawnBytesPerTick` → Match World 的 `NetEntry::SpawnBytesPerTick`。

### 第 2 步 `SearchItems` 與漏斗

- `SearchItems`（權威，FixedUpdate/**Last**）：整理（root 不再是搜的對象、或件的最外層 holder 變了 → 忘掉）；E 在搜的對象上開始（換掉原來的）；打斷（死、holder 不再是搜的對象、離開距離）；到時間翻出下一件（格序＋前序，一步最多一件）；`next == 0` 時有人放新件進去 → 照樣等 `seconds`。
- 漏斗（`MoveItems`）：`MovePlayers` 的 Query 加 `Read<Searching>`、`Write<Revealed>`（參數仍 15 個）。actor 正在搜的 holder 的樹，在一步之內用 `MoveStep::searched` 快取（同一步兩人拿、先拿再整個撿起都看同一棵）。`Reach`：自己的樹／搜的樹已翻出／搜的樹未翻出／都不是。檢查順序照宣告 4.5：還沒翻出 → `NotRevealed`（排在 `OutOfReach` 之後、`NoSuchSlot` 之前）。放進搜的樹的件（搬、拆疊新生的）同一步加進放的人的 `Revealed`。
- `PickUp`：搜的對象只有正在搜它的 actor 撿得起（Q1 C）。
- 拒絕原因 `NotRevealed = 11`（加在最後；「0＝成功、其餘＝原因＋1」不動）。

### 第 3 步 可見性與 Client

- `ShowPlayers`：容器裡的件，最外層 holder 是玩家 → 照 I4-move（不是自己的就藏）；最外層 holder 不是玩家（地上的容器）→ 這個連線的玩家的 `Revealed` 有 `(root, 件)` 才看得到，並 `ShowPrivate<Stack>`（看得到數量）。
- Client 提示（`GroundView.cpp`）：焦點是地上的容器、自己沒在搜它 →「[E] 調べる 名字」；正在搜它 → 照舊「[E] 拾う」／「持ちきれない」。

### 第 4 步 量測

`tests/object_fps_pvp/SearchBudget.cpp` → `gyo_object_fps_pvp_search_budget`（手動跑、不是 ctest）。結果：主 checkout `build/evidence/v8-arch-gyo2-inventory-i4-search/budget.txt`（這台 Intel Mac，2000 幀、暖機 300 幀）。

| 情境 | T1 三個 System p99 | T2 ReplicateOut 平均 | 每 Peer 下行 p99 | 備註 |
|---|---|---|---|---|
| S-a 8 人、8 箱、不搜 | 343.8 µs | 288.8 µs | 58 B | 基準 |
| S-b 1／2／4／8 人搜同一箱 | 95.8／132.5／215.9／331.6 µs | 54.3／72.9／102.1／159.1 µs | 811 B | 一 tick 一件，每 45 tick 清掉 `Revealed` 重翻 |
| S-c 8 人各搜一箱 | 651.0 µs | 404.6 µs | 811 B | |
| S-d 1006 件、8 人 | 848.4 µs | 1513.1 µs | 58 B | 進場 16 幀全部送到（第一個 Peer 到那時共 32336 B）；延後的 spawn 5040 個、最長等 6 tick |
| S-e S-b 8 人 N2＝0 | 303.7 µs | 143.6 µs | 811 B | |
| S-e S-d N2＝0 | 895.5 µs | 1380.4 µs | 58 B | 進場 10 幀（59079 B） |

- T1（≤ 1.56 ms）、T2（≤ 3.9 ms）、T4（≤ 58＋2048 B）、T5（16 ≤ ⌈32336 ÷ 2048⌉＋2＝18）都在門檻內。T5 用的是「到那時送出的總位元組」，比新實體的位元組大，所以是較鬆一側的估計。
- T3（每 tick 新實體的位元組 ≤ 2048＋最大的一個實體）**沒有直接量到**：量測只看得到每 Peer 的總下行；進場那 16 幀平均每幀約 2021 B，和上限一致，但不是逐 tick 的新實體位元組。N2 的逐 tick 契約由 net 的測試（#415）守。
- 看到的趨勢：`ShowPlayers` 每幀重算，1000 件時 8 個 Peer 約 570 µs（佔 T1 的大半）。在門檻內；宣告第 6.3 節列的「只在有變化時重算」是之後超過時的方向。
- 「每 tick」實際是「每幀」：一幀 16 ms、一步 15.625 ms，偶爾一幀兩步。

### 核心 PvP 改前改後

改前 `746e9c8b8`（暫時 worktree）、改後本工作樹，同一台 Mac，`--report --check` 都 exit 0（`build/evidence/v8-arch-gyo2-inventory-i4-search/core_ab.md`）：

- `res` 行 16868 行逐行相同；`coverage` 行相同；`own`、`land`、`fall`、`lone` 行相同。
- 不同的：`rest`、`net`、`local` 行（權威 digest：每個玩家多了 `Searching`、`Revealed`）；`report` 多了兩個複製 component、`SearchItems`、dataset type 19／20，protocol hash `69908132508121ff` → `cebbdf817910eb3b`。都是宣告第 7 節預期的。
- 核心腳本的 Match 不讀 `match.json`（N2＝0），N2 的影響由量測（S-d、S-e）看。

### 和宣告不同的地方（實作時的判斷）

- `SearchItems` 放在 FixedUpdate 的 `Last`，不是 `PostUpdate` 裡 `MoveItems` 之後（宣告 4.2、9.3「排在 `MoveItems` 之後」的意思不變，只是跨過一個同步點）。原因：Kernel 不自動插同步點，`MoveItems` 的指令（`ItemIn` 的變更）在 stage 結尾才套用；同在 `PostUpdate` 時，`SearchItems` 讀到舊的 `ItemIn`，把放的人剛加進 `Revealed` 的件當成「root 變了」清掉（`[pvp-i4s-put-unrevealed]` 失敗才發現）。放到下一個 stage 後讀到套用後的位置；連帶 Q1 C 的整個撿起在同一步就停搜。
- 量測程式的執行檔照同組名字叫 `gyo_object_fps_pvp_search_budget`（宣告寫 `object_fps_pvp_search_budget`）。
- 宣告 4.8 的拒絕文字 `refusal.item.not_revealed`：gyo2 現在還沒有 Client 的物品拒絕文字表（卡 1 的範圍），本批沒有加。交卡 1／I4-ui。
- 測試：`ItemRequestTests` 的共用部分搬到 `ItemTestSupport.hpp`（`SearchTests` 共用）；測試自己組的玩家補 `Searching`、`Revealed`（和 Match 生成的玩家一樣）；`Session` 可以帶 `WorldOptions` 的調整（N2 開關）。

### 第 5 步 merge gyo2

衝突兩處：`match_main.cpp` 的 `WorldOptions`（本批的 `spawnBytesPerTick` 與 gyo2 的 `expedition` 照欄位順序並排）；`mutations.json`（兩邊在檔尾各加條目，照 id 合併，1039 條）。之後完整建置、`ctest -L "cpu|shader"` 309/309 通過。

### 第 5 步 審查之後的修正（宣告修訂 8）

設計審查（Opus／high，general-purpose；給宣告與 git 範圍 `640120209..964ff4af5`）沒有 blocker。照改的：

| # | 指出 | 處理 |
| --- | --- | --- |
| 1 | 同一步「整個撿起再丟下」：`SearchItems` 在 Last 看不到中間狀態，別人的 `Revealed` 留著，丟回地上後不必重翻 | 先照建議在漏斗清（`ForgetHolder`），補的測試卻顯示：那一步之後背包**同時有 `ItemIn` 和 `OnGround`**。Kernel 的同步點先套所有 Remove 再套所有 Insert（`engine/ecs/kernel/src/World.cpp:1000`、`:1120`），同一步撿起又 `Drop` 的件兩個都留下——I4-move 起就有、任何件都會的缺陷。改成漏斗拒絕「這一步才從地上撿起的件」的 `Drop`（`OutOfReach`），`ForgetHolder` 拿掉（撿起後 `SearchItems` 照舊停、忘）。測試「a pack picked up is not dropped in the same step…」`[pvp-i4s-drop-taken]`，突變 `pvp-i4s-drop-taken`。交主會話：I4-move 的缺陷 |
| 2 | 放進搜的容器時，格裡原有的件沒翻出也照樣合併（放的人的件併進看不到的疊）或回 `SlotTaken`（透露那格有東西） | 回 `NotRevealed`（排在 `BadCount` 之後、`SlotTaken` 之前）。`[pvp-i4s-put-on-unrevealed]`，突變同名 |
| 3 | 檔頭註解寫 PostUpdate | 改成 Last，宣告補修訂 8 |
| 4 | N2 的接線只看資源，沒看行為 | 加：限制設成 256 時進場的 `spawnsDeferred > 0`、不設時 0（`[pvp-i4s-spawn-budget]`）。`match_main` 把 `MatchConfig` 填進 `WorldOptions` 那一行和 `handInTimeoutSeconds` 同寫法，不另抽函式 |
| 6 | Q1 C 在「持ちきれない」時沒有測試 | 「a second E at the pack searched that does not fit…」`[pvp-i4s-e-no-room]`：不撿、搜照舊、接著翻下一件 |
| 7 | 宣告第 7 節的位置和實際不一致 | 宣告修訂 8 第 (4) 點 |

不改：5（T3）——要量每 tick 新實體的位元組得動 net Module（宣告第 9.2 節第 5 條）；6 的另外兩項（Client 層看「自己放的」、A 拿走之後的可見性）由 Match 層的 `Revealed` 判定與 I4-move 的可見性測試守，記為缺口。

純淨 Code Review（Fable 5.2／high，`pure-code-reviewer`；prompt 只給範圍 `640120209..964ff4af5`，只從 git 讀）沒有確定的 bug。

本批照改：

| # | 指出 | 處理 |
| --- | --- | --- |
| 1 | 「E 對容器是搜還是撿」分寫在 `MoveItems`、`SearchItems`、Client 提示三處，靠 stage 先後成立 | 共用 `EStartsSearch`（`Search.hpp`），E 只由 `MoveItems` 處理：開始搜寫 `Searching{holder, 0}`（`MovePlayers` 的 `Searching` 改成 `Write`），`SearchItems` 不讀 `Interacted`、照 `next == 0` 設時間（時間不變）。不這樣改時，`MoveItems` 撿起的那個 E 會被 `SearchItems` 在下一個 stage 再讀一次（新測試抓到）。突變 `pvp-i4s-no-start` |
| 3（部分） | `PickUp` 直接解參考 `Get<Searching>`，actor 不一定有 | `EStartsSearch` 收指標，沒有時當成沒在搜 |
| 4 | `order` 讀檔後沒寫進規則、`SearchOrderOf` 不讀它 | parser 寫入，`SearchOrderOf` 依它分派（現在只有 `Slots`） |
| 5（部分） | 同一個 predicate 寫兩次、每步先算翻出順序、`rootOf` 沒有層數上限 | 取名 `stale`；時間沒到不算順序；`rootOf` 最多走 `kMaxCarriedDepth` 層 |
| 6（部分） | `Searched` 讀起來像「已搜過」；`Reach` 和專案裡的距離撞名、帶 flag 參數 | `Searchable`；`ItemAccess`，拆成 `accessToItem`／`accessToHolder` |
| 11（部分） | `kItemRefusals = 12` 要手動同步；接線測試寫死 2048 | 從最後一個 enumerator 推出；N2 的行為測試用任意值 256 |

交主會話（結構，影響範圍大於本批）：

| # | 指出 | 我的看法 |
| --- | --- | --- |
| 2 | GroundItems 與 Search 互相依賴；held tree（`HeldTree` 等）關在 `GroundItems.cpp`，搜的那邊重建一次 | 同意。和 I4-move 純淨 Code Review 第 1、4～6、8、11 點（`PlanMove`、樹的走訪、拆檔）是同一張重構卡：held tree 獨立成最下層 |
| 3 | 玩家的 component 由兩個生成點與四個測試 fixture 各自手抄 | 同意，一個 player bundle 的出處。不只本批的兩個 component，所有玩家 component 都是這樣，另開 |
| 8 | `Revealed` 用無名 pair，旁邊 `ShowPlayers` 的 pair 方向相反 | 同意，具名 struct；牽動 codec，和 2 一起 |
| 9 | `Revealed`、`Searching.next` 複製到 Client，production 沒有讀者；`Revealed` 每次變動整個重送 | I4-ui 用 `Searching`（進度）；`Revealed` 要不要送，交 I4-ui 判斷（Client 可以從「件有沒有送來」知道翻出了什麼） |
| 10、13 | `Carry` 混三件事；測試的 `Session` 參數過多、`SearchBudget` 的情境分支 | 同 2 的重構卡；測試結構另記 |
| 12 | `spawn_bytes_per_tick` 不能寫「不限制」 | 宣告 4.7 定「正整數、必填」，照宣告 |

## 改判定的檢證（交使用者確認；宣告第 9.2 節第 2 條）

### A. 宣告第 7 節的改判定（宣告寫在 `PickupTests.cpp`，實際在 `ItemRequestTests.cpp`）

兩個案例：「E picks up a pack on the ground…」（改名為「E at a pack on the ground searches it; E again while searching picks it up…」）、「a Match and two Clients: what is inside a pack…」裡 B 撿起背包那段。

① 守的性質：地上的容器連內容整個到撿的人的樹、內容的 `ItemIn` 不動、放法照 `PlanPickup`。
② 緩的面：第一次 E 不再撿（改成開始搜）。
③ 緊的面：第一次 E 之後背包還在地上、`Searching.holder` 是它（兩處都 `REQUIRE`，第一案標 `[pvp-i4s-e-picks]`）。
④ 緩的部分由 `SearchTests` 的「E at a pack…」與「a search stops…」守（`[pvp-i4s-e-picks]` 第一次 E 只開始搜、`[pvp-i4s-e-picks-whole]` 第二次 E 整個連內容撿起）；第二次 E 之後的判定逐字不變。
⑤ 證據：`ItemRequestTests.cpp` 的 diff；本機 `world: item requests*` 通過。

### B. 超出第 7 節：拒絕原因的邊界（`HandInTests.cpp`「the codecs read back what they write…」）

① 守的性質：「0＝成功、其餘＝原因＋1」；不認得的拒絕原因讀取失敗。
② 緩的面：「byte 11 讀得到、byte 12 讀不到」→「byte 12 讀得到、byte 13 讀不到」。原因：宣告 4.5 加了第 12 種原因 `NotRevealed`（值 11，寫成 byte 12）。
③ 緊的面：`NotRevealed` 加進來回的清單；新增 `NotRevealed == 11`（`[pvp-i4s-wire-refusal]`，加在最後、不改前面的值）。
④ 「不認得的讀不到」照舊由 byte 13 守；「0＝成功」的判定（`[pvp-i4m-wire-done-zero]`）不動。
⑤ 證據：`HandInTests.cpp` 的 diff；本機通過。

### C. 超出第 7 節：守恆測試的 (f)（`PickupTests.cpp`「conservation over a random play」）

① 守的性質：Client 有 Match 有的件、在同一個位置；別人的樹裡的件 Client 上沒有；物品守恆（(a)～(e)、(g) 不動）。
② 緩的面：(f)「容器裡的件，最外層 holder 不是自己 → Client 上沒有」→ 加例外「最外層 holder 在地上、而且翻給了自己 → Client 上要有，位置同 Match」。這就是宣告 4.6 的設計（翻出的件只給翻出的人看）。
③ 緊的面：那些件原本只檢查「沒有」，現在檢查「有、而且 holder 相同」；隨機操作加「搜中拿（翻出或沒翻出的）」「放進正在搜的容器」，守恆 (a)～(g) 照樣每步檢查。
④ 「別人的樹裡的件看不到」仍由 (f) 檢查；「只給翻出的人」由 `SearchTests` 可見性段 `[pvp-i4s-show-all]`、`[pvp-i4s-reveal-shared]`、`[pvp-i4s-show-revealed]` 守。
⑤ 證據：`PickupTests.cpp` 的 diff；本機通過。另外 (f) 之前先把兩人的搜停掉再跑 60 幀：搜還在進行時，最後幾 tick 才翻出的件 Client 還沒收到（本機實測一次：Match 的 `Revealed` 3 項、Client 2 項），這是測試的時機，不是判定。

### 不是改判定的測試改動

- `ConfigTests`（`match.json` 第 2 版的壞資料）、`RuleLayerTests`（digest 案例的規則資料夾補 `search`、必填清單加 `search`）、`InventoryRulesTests`（`search_rules.json`）：宣告第 8.1 節列的新判定。
- `mutations.json`：`Carry` 改寫、`Config` 版本檢查、提示那行改了位置的 5 條突變更新 `find`（`pu-prompt-fits-ignored`、`sv-config-version-unchecked`、`pvp-i4m-no-ledger`、`pvp-i4m-no-cycle`、`pvp-i4m-no-depth`）；新加 15 條 `pvp-i4s-*`（第 5 步跑）。

## 驗證（本機 macOS x86_64，`test` preset）

- 完整建置無錯誤；`ctest -L "cpu|shader" -j4`：307/307 通過（含 `object_fps_pvp.world`、`client`，`world: search*` 8 案）。
- merge gyo2 之後：`ctest -L "cpu|shader" -j4` 309/309。審查修正之後：309/309；核心 PvP 再跑一次（`core_after2.txt`），`res`、coverage、`own`、`land`、`fall`、`lone` 行仍和改前相同。
- 突變（D184，只跑相關的；log 在主 checkout `build/evidence/v8-arch-gyo2-inventory-i4-search/`）：
  - 第一輪（merge 後，`mut_related.log`）：選出 56 條（新的 15 條、`find` 在本批改動範圍的、殺它的測試被改的）。`pvp-character-not-shown` 的 `cases` 是 `client:*`，整個 client 測試超過 runner 的 300 秒，基準就逾時——它只是因為 `client:*` 也配到本批新的 client 測試才被選進來，拿掉後 55 條：54 killed，`pvp-i4s-no-gone-stop` wrong_failure。
  - 審查修正之後第一次（57 條）：53 killed。`pvp-i4m-wield-in-pack` no_case（它的 `cases` 指的測試在本批改了名，改 `cases`）；`pvp-i4s-keep-root` survived（「件被別人拿走後忘掉」沒有判定在看，在搶同一件的案例補）；`pvp-i4s-no-gone-stop` survived（撿起後沒有碰撞盒，reach 檢查蓋過 `Searchable`，是等價突變，刪掉）；`pvp-i4s-forget-same-step` survived——查出同步點「先 Remove 後 Insert」的缺陷（上表設計審查第 1 點）。
  - 修正之後（`mut_review_fixes.log`，56 條：改到的檔的全部突變、`pvp-i4s-*`、`pvp-i4m-wield-in-pack`）：56/56 killed。
- 交主會話：`pvp-character-not-shown`（`client:*`）在 gyo2 上基準就超過 300 秒。
- 合併前的完整重跑（主會話指示：用 #466 的 `container_run.py` 在 `docker --context gyo-linux` 上跑，不佔本機 build 目錄）：範圍 A（D184 原文，`linux-mutation-declaration` 第 3 節，使用者 2026-12-09 核准）＝`d07f14b91..8651345d7` 的 299 條（`pvp-character-not-shown` 的 `file` 不在 diff 裡，不在範圍內）。種子建置 15 分鐘，3 段（K＝3），299/299 killed，判定有效；單條秒數 world 73、client 101、logic 82。容器與 volume 已 `clean`，交給 I4-death 接著用。證據：主 checkout `build/evidence/i4s-8651345d7/`。
- L1：`8651345d7`（run 48570044785）windows-x64 的警告基準擋下 MSVC C4458（`SearchTests.cpp:52` 的區域變數 `next` 遮住成員），linux-x64、macos-arm64 通過 → 改名 `due`（`6de9af9e8`，完整重跑之後只改了這個名字）。`6de9af9e8`（run 48583036059）：windows-x64 通過；linux-x64 的 `client: departure cutscene: multiplayer: seen late` 偶發失敗（rebuild-batch-plan〈後續小事〉，gyo2 `e170a3eef`），macos-arm64 沒分配到 runner（排隊 15 分鐘後 cancelled）；重跑失敗的 job（第 2 次）：三平台與 CI gate 全部通過。

## 還沒做的（第 5 步與之後）

- 第 5 步：15 條 `pvp-i4s-*` 與相關既有突變、設計審查（Opus／high）、純淨 Code Review（Fable／high）、S12 的狀態、I4 統合 §0.1 例子的修訂（草稿已交使用者看）、L1 三平台、合併前完整突變重跑。
- I4-death 合併後：搜的對象認 `Corpse`、屍體的交互與「調べている」提示、屍體一案的測試。
- 和 I4-death（#476 `10ece7133`）的合併：`ShowPlayers` 裡它加的「最外層 holder 是屍體 → 全部藏」由本批的規則（最外層 holder 不是玩家 → 只給 `Revealed` 有的人）取代，本批後合時拿掉它那條；`MoveItemsSystem` label 由它加（本批不需要）；它的 `RegisterCorpses` 在 NamePlayers 之前、本批的 `RegisterSearch` 在之後；`Rules.cpp` 的 digest 標籤後合的一方再加一。
