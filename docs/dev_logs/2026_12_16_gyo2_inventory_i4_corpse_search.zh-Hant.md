<!-- batch: 2026_12_16_gyo2_inventory_i4_corpse_search -->
# 2026-12-16 翻找認屍體（`v8-arch-gyo2-inventory-i4-corpse-search`）

Owner：「任務卡」翻找認屍體（GYO2 主會話開的卡）。分支 `claude/intelligent-bun-6820e6`（開向 `gyo2`，draft PR #504）。作者 Opus 5.5／high。宣告：[inventory-i4-corpse-search-declaration](../architecture/target/v2/inventory-i4-corpse-search-declaration.zh-Hant.md)（修訂 3）。

## 前提

- 範圍：批次表〈後續小事〉「I4-death 交出去的三件」的 (1)：翻找認得屍體、屍體有 `Interactable` 與碰撞盒（規則的 `interaction.reach`）、提示「調べている」（`prompt.searching`）。
- 下段：wire、protocol hash、屍體的複製形狀都不變。
- 先後：#483 → #503 → 本卡（HANDOFF `v8-arch-gyo2-1212-503-q2-a`）；I4-ui #474 先、本卡後（`-1213-approve-504-start`）。

## 使用者的決定

- **動工前核准**（主會話轉，HANDOFF `v8-arch-gyo2-1213-approve-504-start`）：原話「照建議」。對象＝宣告修訂 2（`53d9890bc`）。Q1＝A：等 Kernel SystemParam 卡（#506，12-13 合併）；和 #474 的先後：#474 先，最後合的一方解衝突；B0 在 #503 合併後開始。
- **開工通知**（主會話，HANDOFF `v8-arch-gyo2-1216-merge-503-502-515`）：#503 已合併（`127f1c2d6`）；同時合了 #502、#515，merge 後先跑建置與相關測試。

## B0：跟上 gyo2、縮 `pvp-character-not-shown` 的 `cases`

- merge `origin/gyo2`（`697ab943e`）→ `acf9c795d`，沒有衝突。
- 基準（只有 merge，本卡的程式還沒放進來）：`cmake --preset test` 全建置通過；`ctest -L "cpu|shader" -j6` 334 個中 332 個通過。`gyo_os_tests`、`os.wake_fallback` 在 -j6 下 60 秒逾時，單獨重跑兩個都通過（0.84 s 起）；Intel Mac 本機負載，和本卡無關。證據：`build/evidence/v8-arch-gyo2-inventory-i4-corpse-search/b0-ctest.log`、`b0-ctest-os-rerun.log`。
- 〈後續小事〉第 166 行：`pvp-character-not-shown` 的 `cases` 從 `client:*` 縮成 `client: it connects*`（殺它的 `ClientTests.cpp:561`，名字以這段開頭的只有這一案）。第一次寫成整個案名，doctest 的 `-tc` 把逗號當分隔，執行器回 `no_case`；改成不含逗號的前綴。基準上 killed，執行器全程 334.6 s（含突變前後兩次重建）。證據：`b0-mutation-character-not-shown.log`。

## B1：世界（認屍體、屍體的格清單、碰撞盒、漏斗與翻找）

1. **屍體的格清單與樹**：`CorpseSlots(rules, corpse)`（`character == 0` → `rules.slots`；其他值 `GYO_ASSERT`，M1 加角色表時改查表）與 `ItemTree::OfCorpse`（深度 0）放在 `world/ItemTree.hpp`，和 `OfPlayer`、`OfGround` 並排。
2. **搜的對象**（`world/Search.hpp`）：
   - `SearchHolders`：Kernel 的具名 struct（#506，`ParamFields`），把「地上的物品」與「屍體」兩個查詢包成一個參數。`MoveItems` 與 `SearchItems` 用它取代原本的地上查詢，`MoveItems` 仍是 16 個參數（宣告 Q1 A 是「等 Kernel 卡」，打包後就不必多一個參數）。
   - `Searchable(rules, holders, id)`：屍體，或地上、定義有容器的物品。
   - `SearchedTreeOf(…)`：屍體 → `OfCorpse`，地上的容器 → `OfGround`。`SearchItems` 的 `OrderOf` 與漏斗的 `SearchedTree` 共用。宣告第 4.1 節寫的是回 `{own, depth}` 的 `SearchedSlots`；兩個呼叫端都拿去建樹，所以直接回樹。
   - `EStartsSearch` 換成 `WhatEDoes(lying, searching, target) → EUse{PickUp, Search, Nothing}`：`lying` 為空表示屍體。伺服器（`PickUp`）與 Client（`GroundItemsOf`）用同一個判斷；屍體正在搜時 → `Nothing`。
3. **漏斗**：`PickUp` 先判 target 是地上的物品或屍體，兩者都不是就不做事；屍體照 `WhatEDoes` 開始搜或不做事，不走 `PlanPickup`。
4. **`PoseCorpses`**（`Corpses.cpp`，兩端，FixedUpdate/First，`RegisterCorpses` 登記）：屍體第一次出現時放 `Transform`、`Collider{Cuboid}`、`Sensor`、`Interactable`，不放 `InteractionReach`。
   - **盒子照死亡動畫最後的姿勢**：宣告第 4.3 節的第 1 步「讀死亡動畫最後一個姿勢」。用暫時的探測測試（不提交）印出 `Death01` 在 0.5／1／2／5／20 秒的命中形狀：2 秒起不再變；身體往後倒，頭在倒下方向約 1.2 m、腳尖在前約 0.27 m；包住全部命中形狀的盒子長約 1.76 m、寬約 0.8 m、高約 0.28 m，中心在倒下方向約 0.5 m。以 `at` 為中心會偏半公尺，所以不採退路。證據：`build/evidence/…/b1-death-pose-probe.txt`。
   - **和宣告不同**：宣告寫「大小用身體資料（長＝身高、寬厚＝2×半徑），中心看動畫決定要不要偏」。實作改成大小與中心都取「死亡動畫最後姿勢的命中形狀的外框」（`CorpseShapeOf`），也就是子彈打得到、Client 畫出來的那個身體；偏移量不寫死在程式裡，換動畫時跟著變。沒有角色（`rules.character` 為空）時才用站立的身體放倒。形狀每個 World 算一次（`Local<KeptCorpseShape>`，角色換了重算）。合併前核准頁列出。
5. **測試**：
   - `ItemTestSupport.hpp`：`LookAt` 拆出 `LookAtPoint`，`Use` 拆出 `UseLooking`（`PlayedMatch` 已有 `Press(id, key, yaw)`，避開同名）。
   - `SearchTests.cpp`：`SearchMatch::LayCorpse`、`UseCorpse`；新增 5 案（開始搜與格序、E 再按不做事、空屍體；打斷（離開距離、開始搜別的、死亡）；翻出的搬、拆、丟，沒翻出的 `NotRevealed`，放進屍體的看得到，樹深到 8 層；`Sensor`、`Interactable`、沒有自己的距離、走得過去；Local World）。
   - `CorpseTests.cpp`：新增 1 案「死亡留下的屍體搜得到」（#503 改好的 `CorpseMatch`，不補 component）。
   - 寫測試時踩到的（測試的錯，不是實作的錯）：第一次把空屍體與 Local World 的屍體擺太遠。視線打到盒子頂的距離約 1.58 m，超過交互距離 1.5 m，E 碰不到；改成和第一案一樣的幾何（屍體在腳前 1 m，打到點約 1.39 m）。
6. **驗證**：全建置通過；`ctest -R object_fps_pvp -L "cpu|shader"` 11/11 通過（`world`、`client.1`～`client.4`、`core_script`、`logic` 等）。證據：`b1-build.log`、`b1-ctest.log`。核心 PvP 的比對（宣告第 6 節）與突變在 B3。

## B2：Client 的提示與可見性

1. **`prompt.searching`**：`UiLine::Searching`（`Search` 之後）、`UiLines.cpp` 的表 `{"prompt.searching", {}, 0}`、`ui/lines.json`「調べている」。
2. **`CorpseSnapshot.searching`**：自己的玩家正在搜這具屍體（`WhatEDoes(nullptr, searching, id) == Nothing`，和伺服器同一個判斷）。
3. **新檔 `src/client/CorpseView.{hpp,cpp}`**：
   - `CorpsesOf`：從 `ClientWorld.cpp` 搬來的屍體 snapshot，加上 `searching`。
   - `ApplyCorpses`：從 `ClientWorld.cpp` 搬來的放屍體，加上 `ShownCorpse{searching}`；兩個 component 都只在變了才寫。
   - `PromptCorpses`（畫面 World，Main/Update，排在 `PromptPickups` 之後，`ShowFocusCard` 的 after 清單加上它）：焦點是屍體時，沒在搜寫 `prompt.search`，在搜寫 `prompt.searching`，資訊行留空。
   - `GroundView.cpp` 的 `OwnHolder` 改名 `OwnPlayerOf`、公開，`CorpsesOf` 共用。
4. **測試**：
   - `FocusCardTests.cpp`（`UiLines`）：`prompt.searching` 讀得到「調べている」；寫了 `{key}` 的被拒。
   - `ClientTests.cpp`：焦點是屍體時「[E] 調べる」，按 E 後「調べている」，兩者都沒有資訊行；拿掉 `prompt.searching` 這一行時動作行是空的，焦點仍是屍體。
   - `SearchTests.cpp`（Match＋兩個 Client）：A 搜屍體，翻出的件只到 A 的 Client；**第 172 行的缺口**：A 把自己格上的釘子放到屍體上，A 的 Client 收到、B 的 Client 不再有（放之前 B 看得到，所以是被藏起來）；A 把翻出的件拿到自己口袋，照 I4-move 的可見性。
5. **和宣告不同**：宣告第 7.1 節寫「A 把翻出的件拿到自己身上後，照 I4-move 的可見性只到 A」。讀 `ShowPlayers`（`PvpWorld.cpp:1574-1580`）後，I4-move 的實際規則是：直接放在玩家格上的件所有連線都看得到（例如手上的槍），只有 `Stack`（數量）是私有的；藏起來的只有容器裡的件，以及地上或屍體樹上的件。第一次照宣告寫「B 收不到」，測試失敗。改成守實際規則：B 的 Client 有這件、holder 是 A，但沒有 `Stack`。實作不改，合併前核准頁列出。
6. **B1 測試的兩處補強**（寫 B3 突變時發現，放在本批一起提交）：
   - **隔著屍體開槍打得到**（宣告第 7.1 節，B1 只測了走過去）：`CorpseTests.cpp` 新增一案。屍體放在架子高度（`at.y = 1.25`），橫躺在 A 打 B 胸口的射線上；先確認射線真的穿過盒子（不然測試會假性通過），再確認 B 一槍死亡。`JudgeShots` 用的是 `Walls`（不含 `Sensor`）。
   - **`pvp-i4cs-corpse-picked` 的抓法**：宣告寫的突變是「搜中按 E 對屍體走撿起」。屍體沒有 `Item`，撿起的路徑會對空指標取值，突變直接崩潰；崩潰不算預期失敗。現在的形狀下唯一看得到的錯誤行為是「搜中按 E 讓屍體重新開始搜」（計時從頭開始），所以突變改成這個。第一案加上「第一件還在計時的時候再按 E，`next` 不變」，原本在全部翻完之後才再按 E，重新開始的結果和原本一樣，抓不到。
7. **驗證**：全建置通過；`ctest -R object_fps_pvp -L "cpu|shader"` 11/11 通過（`b2-build.log`、`b2-ctest.log`，跑在第 6 點的補強之前）。補強之後只重跑了相關段：`world: search*` 16/16、`world: corpses*` 10/10。

## B3：審查（`acf9c795d..bcbf7e2cb`）

兩個審查都只從 git 讀 `bcbf7e2cb`（同時有突變執行器在暫改工作樹）。

- 設計審查：Opus／high，子 Agent，給 diff 與本卡宣告。
- 純淨 Code Review：Opus／high，`pure-code-reviewer`，只給 git 範圍。沒有用 Fable，因為這是遊戲層功能，不是機制級別。

兩邊都沒有 blocker。設計審查認為沒有加守衛、沒有繞過機制，屍體的分支收在 `Searchable`、`SearchedTreeOf`、`WhatEDoes`、`PickUp` 的判斷、`OfCorpse`／`CorpseSlots`、Client 的 `CorpseView`，沒有散開；dev_log 列的和宣告不同的四處都合理。

處理（「純」＝純淨 Code Review，「設」＝設計審查）：

| 指摘 | 來源 | 處理 |
|---|---|---|
| `WhatEDoes` 用 `lying == nullptr` 表示屍體；「是不是 holder」和 `Searchable` 各判一次、判法不同 | 純 should、設 nit | 改：holder 只由 `Searchable` 決定，呼叫端把算好的結果傳進來，不再用空指標表示種類 |
| `CorpseSnapshot.searching` 用「E 沒反應」反推「正在搜」，和 `ShownGroundItem::search` 語意相反 | 純 should、設 nit | 改：直接比 `Searching::holder == id` |
| `OwnPlayerOf`（本批把私有的 `OwnHolder` 公開）和既有的 `world::OwnPlayer` 重複、判法不同 | 純 should、設 should | 改：`CorpsesOf`、`GroundItemsOf` 都用 `PW::OwnPlayer`，刪掉 `OwnPlayerOf` |
| 盒子照死亡姿勢算（和宣告不同的主要一點）沒有測試守；朝錯方向偏、退回放倒的站姿，測試都會過 | 設 should | 改：加一條外部測試（yaw 取非軸向值，死亡最後姿勢的每個命中形狀端點都在盒子裡），加突變「一律走退路」 |
| 形狀快取以 rig 指標失效，但已放的屍體不重放；沒有角色時 `rules.body` 改了不重算 | 純 should、設 nit | 改：一個 World 的規則固定，形狀只算一次，拿掉失效判斷 |
| `PickUp`、`EUse`、`WhatEDoes` 的名字把按鍵「E」寫進 world 層；同層已有 `kPressInteract`、`Interacted`、`Interactable` | 純 should | 改：照 `Interact` 這組用語改名 |
| 角色編號：`CorpseSlots` 有 assert，`CorpseShapeOf` 完全不看 `corpse.character` | 純 nit→should | 改：兩處共用同一個「角色編號 → 角色」的地方 |
| 「死亡最後的姿勢」由 world 層自己湊動畫輸入 | 純 nit | 改：放到 character 模組（由擁有動畫語意的一方回答），world 只取命中形狀 |
| 沒有角色時的退路盒子以腳為中心、往前後各延伸半個身高 | 純 nit | 改：往倒下的方向偏 |
| 焦點卡的提示 System 靠手寫的 after 清單排順序；可以用 SystemSet | 純 nit | 不在本卡：這是 #473 留下的既有模式，列進待開卡清單 |
| `SearchHolders` 的 `ground` 包含所有地上物品，名字比內容窄 | 設 nit | 不改：名字指「搜的對象從哪裡找」，`ground` 欄位就是地上物品的查詢 |
| 測試：視線計算重複三份、`1.5707964F` 和 `pi/2` 寫法不一、`1.61F` 綁住目前盒子的尺寸 | 純 nit | 改：抽出 `LookFrom` helper、統一常數、`1.61` 改成從規則距離算出 |
| 測試：手選的 entity id | 純 nit | 不改：照既有測試的慣例（`6'500'001` 等） |
| Client 的 Sim World「沒有 `InteractionReach`」只在權威端驗過 | 設 nit | 不加：兩端跑同一個 `PoseCorpses`，Client 的焦點測試已證明有 `Interactable` |

暫停：主會話在 12-16 要求本機暫停重工作（使用者要用本機）。當時 12 條相關突變跑到一半，執行器已停，被暫改的 `Search.hpp` 已還原，log 是空的，沒有留下結果。恢復後先照上表修改，再從頭跑突變。

### 審查修改（恢復後）

主會話通知恢復，同時要求收斂本機並行數：ninja -j4、ctest -j4、突變一次一條。

- `WhatEDoes`／`EUse` 改成 `InteractKindOf(searchable, lying, searching, target)`／`InteractKind`。holder 只由 `Searchable` 決定；地上物品的部分抽成 `SearchableItem(rules, definition)`，`Searchable` 和 Client 的 `GroundItemsOf` 共用。`MoveItems` 的 `PickUp` 改名 `Interact`，「既不是地上物品也搜不了」的提前 return 併進 `InteractKindOf` 的 `Nothing`。
- `CorpsesOf` 的 `searching` 直接比 `Searching::holder == id`。
- 刪掉 `OwnPlayerOf`，`CorpsesOf` 與 `GroundItemsOf` 都用 `PW::OwnPlayer`。`CorpseView.cpp` 仍 include `GroundView.hpp`，因為排順序要用 `PromptPickupsSystem`。
- `CharacterOf(rules, corpse) → {slots, rig}`（`ItemTree.hpp`）：`CorpseSlots` 和 `PoseCorpses` 都從它取。只有角色 0 的 assert 現在只在這裡。
- `character::FinalDeathPose(rig)`：死亡最後姿勢的動畫輸入移到 character 模組。`CorpseShapeOf(rig, body)` 只取命中形狀算外框。
- 形狀每個 World 只算一次（`KeptCorpseShape` 只留 `shape`）。
- 沒有角色時的退路盒子：中心 `(0, r, -h/2)`，從腳往後倒。
- 測試：
  - `WorldTestSupport.hpp` 加 `LookFrom(eye, point)`，`LookAtPoint` 與本卡新寫的三處改用它（I4-search 原有的兩處不動）。
  - `1.5707964F` 改成 `pi/2`。
  - 「離開距離」不再寫死 `1.61`：讀屍體的 `Transform` 與盒子，把眼睛放在離盒子「規則距離與地上物品距離的中間」。
  - 新增「盒子包住死亡姿勢」：屍體朝 0.7 rad，`FinalDeathPose` 的每個命中形狀放到屍體的位置與朝向後都在盒子裡（`[pvp-i4cs-box-pose]`）。
- 突變：
  - 新增 `pvp-i4cs-box-fallback`（有角色仍走退路）。
  - `pvp-i4cs-corpse-picked`、`pvp-i4s-e-picks`、`pvp-i4cs-own-reach` 的 `find` 跟著新形狀改。
  - 整份清單每條 `find` 剛好出現一次。
- 驗證：
  - `world: search*`、`corpses*`、`pickups*`、`item*`、`inventory*` 77/77 通過。
  - Client 的屍體提示與地上背包提示 2/2 通過。

### 相關突變（審查修改後）

選法：`find` 落在 `acf9c795d..d727d0f54` 改動行上的 13 條（新的 8 條、`find` 改過的 4 條、`pvp-i4s-reach-any-search`）。一次一條，重建 `CMAKE_BUILD_PARALLEL_LEVEL=4`。**13/13 killed**，約 45 分鐘。證據：`b3-mutations.log`。之前因本機暫停中斷的那一次沒有結果，不算。

全建置與 `ctest -R object_fps_pvp -L "cpu|shader" -j4`：11/11 通過（`b3-build.log`、`b3-ctest.log`）。

### 核心 PvP 改前改後（宣告第 6 節）

before `acf9c795d`、after `d727d0f54`，三個 arena，一般輸出與 `--report`：**整場逐位元相同**（含 digest、協議 hash、登記）。keep 對 before 從第一次死亡那一步起不同，所以腳本確實留下屍體。

和宣告預期不同：宣告預期 digest 從第一次留下屍體那一步起不同、`--report` 多 `PoseCorpses`。實際上權威 dataset 只收權威登記的 component 和寫它們的系統；`PoseCorpses` 放的 `Transform`、`Collider`、`Sensor`、`Interactable` 不在裡面（`PoseGroundItems` 也一樣），所以不進 digest、不在報告。宣告的前提錯了，結果比預期嚴格。這算停止條件第 3 條，原因已查清，記在核准頁。證據：主 checkout `build/evidence/v8-arch-gyo2-inventory-i4-corpse-search/ab/`（`README.zh-Hant.md`）。

### 完整突變重跑（範圍 A，Linux 主機）

照主會話排的順序（兩個 seed 結束後第一個），`container_run.py`：`plan --scope changed-files`（`46168d84b..8e8e083d8`，288 條：object_fps_pvp 287、performance_overlay 1），`start --seed-jobs 4 --seed-cpus 4 --seed-memory 8 --segments 2 --segment-cpus 2 --segment-memory 4`。seed 建置約 37 分鐘，兩段約 3.5 小時。

結果 **VALID：287 killed、0 survived、0 stale、1 `wrong_failure`**（`fc-pickup-info-without-action`）。這條是焦點卡的突變，#483 的完整重跑在 head 與 gyo2 基點都已是 `wrong_failure`（〈後續小事〉第 191 行，觸發是「下一個在 Linux 跑到焦點卡突變的批：保留完整輸出」）。這次照做：用本卡第 0 段的 volume 單獨重跑這一條（2 CPU、不開網路），Linux 上測試 SIGSEGV，doctest 只印 `test case CRASHED`，沒有 `[pvp-focus-card-no-lines]`。原因是突變刪掉 `if (!action)` 整段後解參考空的 `std::optional`；Mac 上讀到空字串而走到 CHECK，所以 Mac 算 killed。是突變寫法的問題，不是程式或測試的問題；改法寫在核准頁第 5 節，交主會話。

跑完 `clean`：本次的容器與 volume 都是 0。證據：主 checkout `build/evidence/i4cs-full/`（`summary.txt`、`fc_pickup_linux_probe.log`、`clean.log`）。L1 三平台（`8e8e083d8`，run 49787034010）通過。

### merge gyo2（#505、#521 之後）

主會話核對時 `merge-tree` 對 `origin/gyo2` 不乾淨，照指示 fetch＋一般 merge（`f7bacef22`）。衝突只在 `games/object_fps_pvp/docs/mutations.json`：本卡與 #521 都在清單尾端加突變，兩邊都留；JSON 照原格式、id 不重複、1131 條的 `find` 都正好一次。`ClientWorld.cpp`、`ClientTests.cpp` 自動合併。

本機（-j4）：建置通過；`ctest -R "object_fps_pvp|kernel|world_inspection" -L "cpu|shader" -j4` 74/74。D184 受影響的突變：`find` 落在兩邊都改的 `ClientWorld.cpp` 改動行上的 1 條、殺它的測試在 `ClientTests.cpp` 被任一方改過的 7 個 TEST_CASE 裡的 21 條（重疊 1 條），共 22 條，一次一條，**22/22 killed**。第一次漏了 `--catalog`，執行器找不到預設清單就結束，沒跑任何突變，補上重跑。完整重跑照主會話指示不再上 Linux。證據：`b4-build.log`、`b4-ctest.log`、`b4-mutations.log`、`b4-mutation-ids.txt`。
